#ifdef WIN32
#include <windows.h>
#endif

#if defined(WIN32) || defined(linux)
#include <GL/gl.h>
#include <GL/glut.h>
#elif defined(__APPLE__)
#include <OpenGL/gl.h>
#include <GLUT/glut.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef WIN32
#define strcasecmp _stricmp
#endif

#include <imageIO.h>
#include <cmath>

#define MAX_TRIANGLES 20000
#define MAX_SPHERES 100
#define MAX_LIGHTS 100

char *filename = NULL;

// The different display modes.
#define MODE_DISPLAY 1
#define MODE_JPEG 2

int mode = MODE_DISPLAY;

#define WIDTH 640
#define HEIGHT 480

// The field of view of the camera, in degrees.
#define fov 60.0

// Buffer to store the image when saving it to a JPEG.
unsigned char buffer[HEIGHT][WIDTH][3];

struct Vertex
{
  double position[3];
  double color_diffuse[3];
  double color_specular[3];
  double normal[3];
  double shininess;
};

struct Triangle
{
  Vertex v[3];
};

struct Sphere
{
  double position[3];
  double color_diffuse[3];
  double color_specular[3];
  double shininess;
  double radius;
};

struct Light
{
  double position[3];
  double color[3];
};

Triangle triangles[MAX_TRIANGLES];
Sphere spheres[MAX_SPHERES];
Light lights[MAX_LIGHTS];
double ambient_light[3];

int num_triangles = 0;
int num_spheres = 0;
int num_lights = 0;

double zeroes[3] = {0, 0, 0};

void plot_pixel_display(int x, int y, unsigned char r, unsigned char g, unsigned char b);
void plot_pixel_jpeg(int x, int y, unsigned char r, unsigned char g, unsigned char b);
void plot_pixel(int x, int y, unsigned char r, unsigned char g, unsigned char b);

int get_sphere_intersection(double origin[3], double view_ray[3], double *final_t);
int get_triangle_intersection(double origin[3], double view_ray[3], double *final_t, double *final_alpha, double *final_beta, double *final_gamma);
bool shoot_shadow_ray(double intersection[3], int light);

void draw_scene()
{
  // Get aspect ratio and FOV in radians
  double aspect_ratio = (double)(WIDTH) / (double)(HEIGHT);
  double field_of_view = (fov * M_PI) / 180.0;

  // Compute image plane bounds at z = -1
  double top = tan(field_of_view / 2.0);
  double bottom = -top;
  double right = aspect_ratio * top;
  double left = -right;

  // Iterate through each pixel
  for (unsigned int x = 0; x < WIDTH; x++)
  {
    glPointSize(2.0);
    glBegin(GL_POINTS);
    for (unsigned int y = 0; y < HEIGHT; y++)
    {
      // Convert pixel at (x, y) to cooresponding spot on image plane
      double u = (double)x / (WIDTH - 1);
      double v = (double)y / (HEIGHT - 1);

      // Find world space coordinates
      double new_x = left + u * (right - left);
      double new_y = bottom + v * (top - bottom);

      // Create a ray of length 1 from (0, 0, 0) to (new_x, new_y, -1)
      double view_ray[3] = {new_x, new_y, -1};

      // Normalize it
      double len = sqrt(new_x * new_x + new_y * new_y + 1);
      view_ray[0] /= len;
      view_ray[1] /= len;
      view_ray[2] /= len;

      // Test for sphere and triangle intersections
      double sphere_hit_t;
      int sphere_hit = get_sphere_intersection(zeroes, view_ray, &sphere_hit_t);
      double triangle_hit_t;
      double alpha, beta, gamma;
      int triangle_hit = get_triangle_intersection(zeroes, view_ray, &triangle_hit_t, &alpha, &beta, &gamma);

      // Store colors
      unsigned char r, g, b;

      // Test for a sphere hit in front of triangle hit
      if (sphere_hit != -1 && (sphere_hit_t < triangle_hit_t))
      {
        // Get data from sphere
        Sphere sphere = spheres[sphere_hit];
        double sphere_x = sphere.position[0];
        double sphere_y = sphere.position[1];
        double sphere_z = sphere.position[2];
        double sphere_r = sphere.radius;

        // Calculate the intersection point
        double intersection[3] = {
            view_ray[0] * sphere_hit_t,
            view_ray[1] * sphere_hit_t,
            view_ray[2] * sphere_hit_t};

        // Calculate the normal at that point
        double normal[3] = {
            (intersection[0] - sphere_x) / sphere_r,
            (intersection[1] - sphere_y) / sphere_r,
            (intersection[2] - sphere_z) / sphere_r};

        // Calculate initial color
        double color[3] = {
            ambient_light[0] * sphere.color_diffuse[0],
            ambient_light[1] * sphere.color_diffuse[1],
            ambient_light[2] * sphere.color_diffuse[2]};

        // Looping over each light to add specular and diffuse
        for (int i = 0; i < num_lights; i++)
        {
          // Shoot a shadow ray to check if the point is in shadow
          double shadowOrig[3] = {
              intersection[0] + normal[0] * 1e-4,
              intersection[1] + normal[1] * 1e-4,
              intersection[2] + normal[2] * 1e-4};
          if (shoot_shadow_ray(shadowOrig, i))
          {
            continue;
          }
          // Calculate L (direction from point to light)
          double L[3] = {
              lights[i].position[0] - intersection[0],
              lights[i].position[1] - intersection[1],
              lights[i].position[2] - intersection[2]};

          // Normalize it
          double len = sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
          L[0] /= len;
          L[1] /= len;
          L[2] /= len;

          // Calculate L dot N
          double L_dot_n = L[0] * normal[0] + L[1] * normal[1] + L[2] * normal[2];
          if (L_dot_n < 0)
          {
            L_dot_n = 0;
          }

          // Calculate R (reflection vector)
          double R[3] = {
              2 * L_dot_n * normal[0] - L[0],
              2 * L_dot_n * normal[1] - L[1],
              2 * L_dot_n * normal[2] - L[2]};

          // Calculate L dot N
          double V[3] = {-intersection[0], -intersection[1], -intersection[2]};
          len = sqrt(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]);
          V[0] /= len;
          V[1] /= len;
          V[2] /= len;

          // Calculate R dot V
          double R_dot_V = R[0] * V[0] + R[1] * V[1] + R[2] * V[2];
          if (R_dot_V < 0)
          {
            R_dot_V = 0;
          }

          // Add diffuse and specular components
          color[0] += lights[i].color[0] * (sphere.color_diffuse[0] * L_dot_n +
                                            sphere.color_specular[0] * pow(R_dot_V, sphere.shininess));
          color[1] += lights[i].color[1] * (sphere.color_diffuse[1] * L_dot_n +
                                            sphere.color_specular[1] * pow(R_dot_V, sphere.shininess));
          color[2] += lights[i].color[2] * (sphere.color_diffuse[2] * L_dot_n +
                                            sphere.color_specular[2] * pow(R_dot_V, sphere.shininess));
        }
        // Set the final R, G, B values
        r = (unsigned char)(fmin(1.0, color[0]) * 255);
        g = (unsigned char)(fmin(1.0, color[1]) * 255);
        b = (unsigned char)(fmin(1.0, color[2]) * 255);
      }

      // Test for a triangle hit
      else if (triangle_hit != -1)
      {
        // Get data from triangle
        Triangle tri = triangles[triangle_hit];

        // Calculate the intersection point
        double intersection[3] = {
            view_ray[0] * triangle_hit_t,
            view_ray[1] * triangle_hit_t,
            view_ray[2] * triangle_hit_t};

        // Interpolate x,y,z coordinates of the normals
        double normal[3] = {
            alpha * tri.v[0].normal[0] + beta * tri.v[1].normal[0] + gamma * tri.v[2].normal[0],
            alpha * tri.v[0].normal[1] + beta * tri.v[1].normal[1] + gamma * tri.v[2].normal[1],
            alpha * tri.v[0].normal[2] + beta * tri.v[1].normal[2] + gamma * tri.v[2].normal[2]};

        // Normalize it
        double len = sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
        normal[0] /= len;
        normal[1] /= len;
        normal[2] /= len;

        // Interpolate kd, ks, and shininess as well
        double kd[3] = {
            alpha * tri.v[0].color_diffuse[0] + beta * tri.v[1].color_diffuse[0] + gamma * tri.v[2].color_diffuse[0],
            alpha * tri.v[0].color_diffuse[1] + beta * tri.v[1].color_diffuse[1] + gamma * tri.v[2].color_diffuse[1],
            alpha * tri.v[0].color_diffuse[2] + beta * tri.v[1].color_diffuse[2] + gamma * tri.v[2].color_diffuse[2]};
        double ks[3] = {
            alpha * tri.v[0].color_specular[0] + beta * tri.v[1].color_specular[0] + gamma * tri.v[2].color_specular[0],
            alpha * tri.v[0].color_specular[1] + beta * tri.v[1].color_specular[1] + gamma * tri.v[2].color_specular[1],
            alpha * tri.v[0].color_specular[2] + beta * tri.v[1].color_specular[2] + gamma * tri.v[2].color_specular[2]};
        double shininess = alpha * tri.v[0].shininess + beta * tri.v[1].shininess + gamma * tri.v[2].shininess;

        // Calculate initial color
        double color[3] = {
            ambient_light[0] * kd[0],
            ambient_light[1] * kd[1],
            ambient_light[2] * kd[2]};

        // Looping over each light to add specular and diffuse
        for (int i = 0; i < num_lights; i++)
        {
          // Shoot a shadow ray to check if the point is in shadow
          double shadowOrig[3] = {
              intersection[0] + normal[0] * 1e-4,
              intersection[1] + normal[1] * 1e-4,
              intersection[2] + normal[2] * 1e-4};
          if (shoot_shadow_ray(shadowOrig, i))
          {
            continue;
          }
          // Calculate L (direction from point to light)
          double L[3] = {
              lights[i].position[0] - intersection[0],
              lights[i].position[1] - intersection[1],
              lights[i].position[2] - intersection[2]};

          // Normalize it
          double len = sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
          L[0] /= len;
          L[1] /= len;
          L[2] /= len;

          // Calculate L dot N
          double L_dot_n = L[0] * normal[0] + L[1] * normal[1] + L[2] * normal[2];
          if (L_dot_n < 0)
          {
            L_dot_n = 0;
          }

          // Calculate R (reflection vector)
          double R[3] = {
              2 * L_dot_n * normal[0] - L[0],
              2 * L_dot_n * normal[1] - L[1],
              2 * L_dot_n * normal[2] - L[2]};

          // Calculate L dot N
          double V[3] = {-intersection[0], -intersection[1], -intersection[2]};
          len = sqrt(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]);
          V[0] /= len;
          V[1] /= len;
          V[2] /= len;

          // Calculate R dot V
          double R_dot_V = R[0] * V[0] + R[1] * V[1] + R[2] * V[2];
          if (R_dot_V < 0)
          {
            R_dot_V = 0;
          }

          // Add diffuse and specular components
          color[0] += lights[i].color[0] * (kd[0] * L_dot_n + ks[0] * pow(R_dot_V, shininess));
          color[1] += lights[i].color[1] * (kd[1] * L_dot_n + ks[1] * pow(R_dot_V, shininess));
          color[2] += lights[i].color[2] * (kd[2] * L_dot_n + ks[2] * pow(R_dot_V, shininess));
        }
        // Set the final R, G, B values
        r = (unsigned char)(fmin(1.0, color[0]) * 255);
        g = (unsigned char)(fmin(1.0, color[1]) * 255);
        b = (unsigned char)(fmin(1.0, color[2]) * 255);
      }
      else
      {
        r = 255;
        g = 255;
        b = 255;
      }
      // Plot the pixel
      plot_pixel(x, y, r, g, b);
    }
    glEnd();
    glFlush();
  }
  printf("Ray tracing completed.\n");
  fflush(stdout);
}

int get_sphere_intersection(double origin[3], double view_ray[3], double *final_t)
{
  int closest_sphere = -1;
  double closest_sphere_distance = MAXFLOAT;

  // Iterate through each sphere in the scene, finding the closest intersection
  for (int i = 0; i < num_spheres; i++)
  {
    // Get data from sphere
    double sphere_x = spheres[i].position[0];
    double sphere_y = spheres[i].position[1];
    double sphere_z = spheres[i].position[2];
    double sphere_r = spheres[i].radius;

    // Vector from sphere center to ray origin
    double to_center_x = origin[0] - sphere_x;
    double to_center_y = origin[1] - sphere_y;
    double to_center_z = origin[2] - sphere_z;

    // Calculate a, b, and c
    double a = 1.0;
    double b = 2 * (view_ray[0] * to_center_x + view_ray[1] * to_center_y + view_ray[2] * to_center_z);
    double c = to_center_x * to_center_x + to_center_y * to_center_y + to_center_z * to_center_z - sphere_r * sphere_r;

    // Use quadratic formula
    double inside_sqrt = b * b - 4 * c;
    if (inside_sqrt >= 0)
    {
      double temp = sqrt(inside_sqrt);
      // Calculae t0 and t1
      double t0 = (-b - temp) / 2;
      double t1 = (-b + temp) / 2;
      // Get the closest t
      double min_t = t0;
      if (t1 < t0)
      {
        min_t = t1;
      }
      // Save it as the closest sphere if it is
      if (min_t > 0 && min_t < closest_sphere_distance)
      {
        closest_sphere_distance = min_t;
        closest_sphere = i;
      }
    }
  }
  *final_t = closest_sphere_distance;
  return closest_sphere;
}

int get_triangle_intersection(double origin[3], double view_ray[3], double *final_t, double *final_alpha, double *final_beta, double *final_gamma)
{
  int closest_tri = -1;
  double closest_tri_distance = MAXFLOAT;

  // Iterate through each sphere in the scene, finding the closest intersection
  for (int i = 0; i < num_triangles; i++)
  {
    // Get point data from triangle
    double p1[3];
    p1[0] = triangles[i].v[0].position[0];
    p1[1] = triangles[i].v[0].position[1];
    p1[2] = triangles[i].v[0].position[2];
    double p2[3];
    p2[0] = triangles[i].v[1].position[0];
    p2[1] = triangles[i].v[1].position[1];
    p2[2] = triangles[i].v[1].position[2];
    double p3[3];
    p3[0] = triangles[i].v[2].position[0];
    p3[1] = triangles[i].v[2].position[1];
    p3[2] = triangles[i].v[2].position[2];

    // Get two edges of triangle
    double p1p2[3] = {p2[0] - p1[0], p2[1] - p1[1], p2[2] - p1[2]};
    double p1p3[3] = {p3[0] - p1[0], p3[1] - p1[1], p3[2] - p1[2]};

    // Compute cross product
    double normal[3] = {
        p1p2[1] * p1p3[2] - p1p2[2] * p1p3[1],
        p1p2[2] * p1p3[0] - p1p2[0] * p1p3[2],
        p1p2[0] * p1p3[1] - p1p2[1] * p1p3[0]};

    // Normalize it
    double len = sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    normal[0] /= len;
    normal[1] /= len;
    normal[2] /= len;

    // Calculate n dot d
    double n_dot_d = normal[0] * view_ray[0] + normal[1] * view_ray[1] + normal[2] * view_ray[2];

    // Calculate plane offset
    double d = -(normal[0] * p1[0] + normal[1] * p1[1] + normal[2] * p1[2]);

    // Calculate n dot origin
    double n_dot_o = normal[0] * origin[0] + normal[1] * origin[1] + normal[2] * origin[2];

    // Calculate t
    double t = -(n_dot_o + d) / n_dot_d;

    // Check if they are parallel, behind eye, or farther than previous hit
    if (n_dot_d == 0 || t < 0 || t > closest_tri_distance)
    {
      continue;
    }
    else
    {
      // Find where the ray intersects the triangle's plane
      double intersection[3] = {origin[0] + t * view_ray[0], origin[1] + t * view_ray[1], origin[2] + t * view_ray[2]};

      // Find best 2D plane for projection
      const char *plane = "xy";
      if (fabs(normal[0]) > fabs(normal[1]) && fabs(normal[0]) > fabs(normal[2]))
      {
        plane = "yz";
      }
      else if (fabs(normal[1]) > fabs(normal[2]))
      {
        plane = "xz";
      }

      // Project onto that plane
      double p1u, p1v, p2u, p2v, p3u, p3v, piu, piv;
      if (strcmp(plane, "xy") == 0)
      {
        p1u = p1[0];
        p1v = p1[1];
        p2u = p2[0];
        p2v = p2[1];
        p3u = p3[0];
        p3v = p3[1];
        piu = intersection[0];
        piv = intersection[1];
      }
      else if (strcmp(plane, "xz") == 0)
      {
        p1u = p1[0];
        p1v = p1[2];
        p2u = p2[0];
        p2v = p2[2];
        p3u = p3[0];
        p3v = p3[2];
        piu = intersection[0];
        piv = intersection[2];
      }
      else
      {
        p1u = p1[1];
        p1v = p1[2];
        p2u = p2[1];
        p2v = p2[2];
        p3u = p3[1];
        p3v = p3[2];
        piu = intersection[1];
        piv = intersection[2];
      }

      // Compute areas using barycentric coordinates
      double area_p1p2p3 = 0.5 * ((p2u - p1u) * (p3v - p1v) - (p3u - p1u) * (p2v - p1v));
      double area_pip2p3 = 0.5 * ((p2u - piu) * (p3v - piv) - (p3u - piu) * (p2v - piv));
      double area_p1pip3 = 0.5 * ((p3u - piu) * (p1v - piv) - (p1u - piu) * (p3v - piv));
      double area_p1p2p = 0.5 * ((p1u - piu) * (p2v - piv) - (p2u - piu) * (p1v - piv));

      // Compute alpha beta and gamma
      double alpha = area_pip2p3 / area_p1p2p3;
      double beta = area_p1pip3 / area_p1p2p3;
      double gamma = area_p1p2p / area_p1p2p3;

      // If we are inside the triangle
      if (alpha >= 0 && beta >= 0 && gamma >= 0 && alpha <= 1 && beta <= 1 && gamma <= 1)
      {
        // Check if its the closest triangle
        if (t < closest_tri_distance)
        {
          closest_tri_distance = t;
          closest_tri = i;
          *final_alpha = alpha;
          *final_beta = beta;
          *final_gamma = gamma;
        }
      }
    }
  }
  *final_t = closest_tri_distance;
  return closest_tri;
}

bool shoot_shadow_ray(double intersection[3], int light)
{
  // Calculate L (direction from point to light)
  double L[3] = {
      lights[light].position[0] - intersection[0],
      lights[light].position[1] - intersection[1],
      lights[light].position[2] - intersection[2]};

  // Normalize it
  double len = sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
  L[0] /= len;
  L[1] /= len;
  L[2] /= len;
  // Shoot ray toward the light from the intersection point
  double t;
  double dummy;

  // Check if the ray hits any sphere before the light
  int s = get_sphere_intersection(intersection, L, &t);
  if (s != -1 && t > 1e-4 && t < len)
  {
    return true;
  }

  // Check if the ray hits any triangle before the light
  int tri = get_triangle_intersection(intersection, L, &t, &dummy, &dummy, &dummy);
  if (tri != -1 && t > 1e-4 && t < len)
  {
    return true;
  }

  return false;
}

void plot_pixel_display(int x, int y, unsigned char r, unsigned char g, unsigned char b)
{
  glColor3f(((float)r) / 255.0f, ((float)g) / 255.0f, ((float)b) / 255.0f);
  glVertex2i(x, y);
}

void plot_pixel_jpeg(int x, int y, unsigned char r, unsigned char g, unsigned char b)
{
  buffer[y][x][0] = r;
  buffer[y][x][1] = g;
  buffer[y][x][2] = b;
}

void plot_pixel(int x, int y, unsigned char r, unsigned char g, unsigned char b)
{
  plot_pixel_display(x, y, r, g, b);
  if (mode == MODE_JPEG)
    plot_pixel_jpeg(x, y, r, g, b);
}

void save_jpg()
{
  printf("Saving JPEG file: %s\n", filename);

  ImageIO img(WIDTH, HEIGHT, 3, &buffer[0][0][0]);
  if (img.save(filename, ImageIO::FORMAT_JPEG) != ImageIO::OK)
    printf("Error in saving\n");
  else
    printf("File saved successfully\n");
}

void parse_check(const char *expected, char *found)
{
  if (strcasecmp(expected, found))
  {
    printf("Expected '%s ' found '%s '\n", expected, found);
    printf("Parsing error; abnormal program abortion.\n");
    exit(0);
  }
}

void parse_doubles(FILE *file, const char *check, double p[3])
{
  char str[100];
  fscanf(file, "%s", str);
  parse_check(check, str);
  fscanf(file, "%lf %lf %lf", &p[0], &p[1], &p[2]);
  printf("%s %lf %lf %lf\n", check, p[0], p[1], p[2]);
}

void parse_rad(FILE *file, double *r)
{
  char str[100];
  fscanf(file, "%s", str);
  parse_check("rad:", str);
  fscanf(file, "%lf", r);
  printf("rad: %f\n", *r);
}

void parse_shi(FILE *file, double *shi)
{
  char s[100];
  fscanf(file, "%s", s);
  parse_check("shi:", s);
  fscanf(file, "%lf", shi);
  printf("shi: %f\n", *shi);
}

int loadScene(char *argv)
{
  FILE *file = fopen(argv, "r");
  if (!file)
  {
    printf("Unable to open input file %s. Program exiting.\n", argv);
    exit(0);
  }

  int number_of_objects;
  char type[50];
  Triangle t;
  Sphere s;
  Light l;
  fscanf(file, "%i", &number_of_objects);

  printf("number of objects: %i\n", number_of_objects);

  parse_doubles(file, "amb:", ambient_light);

  for (int i = 0; i < number_of_objects; i++)
  {
    fscanf(file, "%s\n", type);
    printf("%s\n", type);
    if (strcasecmp(type, "triangle") == 0)
    {
      printf("found triangle\n");
      for (int j = 0; j < 3; j++)
      {
        parse_doubles(file, "pos:", t.v[j].position);
        parse_doubles(file, "nor:", t.v[j].normal);
        parse_doubles(file, "dif:", t.v[j].color_diffuse);
        parse_doubles(file, "spe:", t.v[j].color_specular);
        parse_shi(file, &t.v[j].shininess);
      }

      if (num_triangles == MAX_TRIANGLES)
      {
        printf("too many triangles, you should increase MAX_TRIANGLES!\n");
        exit(0);
      }
      triangles[num_triangles++] = t;
    }
    else if (strcasecmp(type, "sphere") == 0)
    {
      printf("found sphere\n");

      parse_doubles(file, "pos:", s.position);
      parse_rad(file, &s.radius);
      parse_doubles(file, "dif:", s.color_diffuse);
      parse_doubles(file, "spe:", s.color_specular);
      parse_shi(file, &s.shininess);

      if (num_spheres == MAX_SPHERES)
      {
        printf("too many spheres, you should increase MAX_SPHERES!\n");
        exit(0);
      }
      spheres[num_spheres++] = s;
    }
    else if (strcasecmp(type, "light") == 0)
    {
      printf("found light\n");
      parse_doubles(file, "pos:", l.position);
      parse_doubles(file, "col:", l.color);

      if (num_lights == MAX_LIGHTS)
      {
        printf("too many lights, you should increase MAX_LIGHTS!\n");
        exit(0);
      }
      lights[num_lights++] = l;
    }
    else
    {
      printf("unknown type in scene description:\n%s\n", type);
      exit(0);
    }
  }
  return 0;
}

void display()
{
}

void init()
{
  glMatrixMode(GL_PROJECTION);
  glOrtho(0, WIDTH, 0, HEIGHT, 1, -1);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  glClearColor(1, 1, 1, 1);
  glClear(GL_COLOR_BUFFER_BIT);
}

void idle()
{
  // Hack to make it only draw once.
  static int once = 0;
  if (!once)
  {
    draw_scene();
    if (mode == MODE_JPEG)
      save_jpg();
  }
  once = 1;
}

int main(int argc, char **argv)
{
  if ((argc < 2) || (argc > 3))
  {
    printf("Usage: %s <input scenefile> [output jpegname]\n", argv[0]);
    exit(0);
  }
  if (argc == 3)
  {
    mode = MODE_JPEG;
    filename = argv[2];
  }
  else if (argc == 2)
    mode = MODE_DISPLAY;

  glutInit(&argc, argv);
  loadScene(argv[1]);

  glutInitDisplayMode(GLUT_RGBA | GLUT_SINGLE);
  glutInitWindowPosition(0, 0);
  glutInitWindowSize(WIDTH, HEIGHT);
  int window = glutCreateWindow("Ray Tracer");
#ifdef __APPLE__
  // This is needed on recent Mac OS X versions to correctly display the window.
  glutReshapeWindow(WIDTH - 1, HEIGHT - 1);
#endif
  glutDisplayFunc(display);
  glutIdleFunc(idle);
  init();
  glutMainLoop();
}
